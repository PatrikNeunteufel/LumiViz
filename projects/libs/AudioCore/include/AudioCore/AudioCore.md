# AudioCore — allgemeines Audio ohne Qt

> **Version:** 0.2.0  
> **Datum:** 2026-12-29  
> **Typ:** CppModuleDoc  
> **Status:** gebaut (Stufe 34e-2)  
> **Modul:** AudioCore (STATIC, `projects/libs/AudioCore`)  
> **Namespace:** `lumi::audio`  
> **Abhängigkeiten:** Standardbibliothek; kein Qt, kein `windows.h`  
> **Zielgruppe:** Entwickler  
> **Sprache:** Deutsch

---

## 1. Zweck

Was Composer, Loop, Export, Freeze, Aufnahme und die Messung gemeinsam brauchen und nicht an ein Instrument gebunden
ist. **ME1 a** (Patrik S177, `docs/audio/Instrumente_IC_Konzept.md` §6): `Loudness` und `WavFormat` kamen aus der App
hierher, nicht in `InstrumentMeasure` — der Composer misst Songs und soll nicht an einer Instrument-Bibliothek hängen
(Kipppunkt von KN1 a). Die App und `InstrumentMeasure` hängen an `AudioCore`; das Paket `audiocore` bleibt für andere Repos
(IC ist seit S182 aufgelöst, TP1 a entfällt). Übernahme: Journal J20.

## 2. Bau

- `Solution.json`: STATIC, `compile_options` nach E1 a wie die Instrument-Bibliotheken (PRIVATE); gerechnet wird in
  den `.cpp`-Dateien.
- `src/Source.cmake` nennt Quellen und Köpfe. Paket `package_audiocore` → `out/package/audiocore-v<ver>.zip`.

## 3. Schnittstellen

| Kopf | Inhalt |
|---|---|
| `Loudness.hpp` | Lautheit nach EBU R128 / ITU-R BS.1770 eines Stereo-Signals: integriert mit beiden Gates, Maximum Momentary (0,4 s) und Short-term (3 s), Spitze (EBU Tech 3341) |
| `WavFormat.hpp` | WAV lesen ohne Qt: RIFF/WAVE, PCM 16/24 Bit, IEEE float 32 Bit, Mono/Stereo, auch `WAVE_FORMAT_EXTENSIBLE` (`readWavBytes`, `readWavFile`); seit 0.2.0 der eigene Block `lvld` (`WavContent::lead`: so viele Frames liegen vor dem Schlag) |

Geschrieben wird WAV weiter mit Qt in der App (`audio/WavFile`: 32/24/16 Bit mit Dither); ein Schreiber ohne Qt (IC
`writeWav`) fehlt hier noch (Journal J20, offen).

## 4. Tests

- `test_ComposerLoudness.cpp` (gegen die Prüftöne aus EBU Tech 3341), `test_ComposerClipLoudness.cpp`, `test_LoopLevel.cpp`.
- `test_WavFile.cpp` (Lesen ohne Qt), die Salamander-Fälle (lesen die Aufnahme über `readWavFile`).

## 5. Changelog

| Version | Datum | Änderung |
|---|---|---|
| 0.2.0 | 2026-12-29 | Session 322 (36-9d). `WavContent::lead` aus dem Block `lvld`, den die App bei eingefrorenen Clips schreibt; andere Programme überspringen ihn. |
| 0.1.1 | 2026-12-21 | Session 299 (34l-4, Doku; Bibliothek 0.1.0). Abgleich mit dem Code und `Solution.json` zum Abschluss der Stufe 34: der Kopf mit harten Umbrüchen, §1 ohne IC als Bezieher; am Code nichts geändert seit 0.1.0. |
| 0.1.0 | 2026-11-08 | Session 177. Angelegt mit 34e-2 (ME1 a): `Lautheit`, `WavFormat` aus der App. |
